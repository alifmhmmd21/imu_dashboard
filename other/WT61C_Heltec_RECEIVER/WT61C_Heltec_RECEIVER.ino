// ============================================================
//  RECEIVER — Heltec LoRa 32 V2
//  Receives IMU data via LoRa, displays on OLED
//  No sensor connected — LoRa only
// ============================================================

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
#define LORA_FREQ  915E6   // must match sender!

// ── Received values ───────────────────────────────────────────
float angleX, angleY, angleZ;
float accX,   accY,   accZ;
float gyroX,  gyroY,  gyroZ;
float temperature;
uint32_t packetCount = 0;
int      rssi        = 0;
float    snr         = 0;
uint32_t lastReceived = 0;

// ── Display page cycling ──────────────────────────────────────
uint8_t  displayPage    = 0;
uint32_t lastPageSwitch = 0;
#define  PAGE_INTERVAL_MS 3000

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

  // LoRa settings — must match sender exactly
  LoRa.setSpreadingFactor(7);
  LoRa.setSignalBandwidth(125E3);
  LoRa.setCodingRate4(5);
  LoRa.setSyncWord(0xF3);

  // Splash
  display.clear();
  display.setFont(ArialMT_Plain_16);
  display.drawString(0, 0, "IMU RECEIVER");
  display.setFont(ArialMT_Plain_10);
  display.drawString(0, 20, "LoRa: OK");
  display.drawString(0, 32, "Waiting for data...");
  display.display();
  delay(1500);

  Serial.println("[OK] Receiver ready, waiting for packets...");
}

// ── Parse received CSV string ─────────────────────────────────
// Format: "R:roll,P:pitch,Y:yaw,AX:ax,AY:ay,AZ:az,GX:gx,GY:gy,GZ:gz,T:temp,N:count"
void parsePayload(String payload) {
  // Helper lambda to extract float after "KEY:"
  auto extractVal = [&](String key) -> float {
    int idx = payload.indexOf(key + ":");
    if (idx == -1) return 0.0f;
    idx += key.length() + 1;
    int end = payload.indexOf(",", idx);
    if (end == -1) end = payload.length();
    return payload.substring(idx, end).toFloat();
  };

  angleX      = extractVal("R");
  angleY      = extractVal("P");
  angleZ      = extractVal("Y");
  accX        = extractVal("AX");
  accY        = extractVal("AY");
  accZ        = extractVal("AZ");
  gyroX       = extractVal("GX");
  gyroY       = extractVal("GY");
  gyroZ       = extractVal("GZ");
  temperature = extractVal("T");
  packetCount = (uint32_t)extractVal("N");
}

// ── Receive LoRa packet ───────────────────────────────────────
void receiveLoRa() {
  int packetSize = LoRa.parsePacket();
  if (packetSize == 0) return;

  String incoming = "";
  while (LoRa.available()) {
    incoming += (char)LoRa.read();
  }

  rssi = LoRa.packetRssi();
  snr  = LoRa.packetSnr();
  lastReceived = millis();

  parsePayload(incoming);
  Serial.println("Recv: " + incoming);
  Serial.printf("RSSI: %d  SNR: %.1f\n", rssi, snr);
}

// ── Check if signal is stale (no packet for 3s) ───────────────
bool isStale() {
  return (millis() - lastReceived > 10000);
}

// ── OLED: Orientation page ────────────────────────────────────
void drawAnglesPage() {
  char line[28];
  display.setFont(ArialMT_Plain_10);
  display.drawString(0, 0, "ORIENTATION  #" + String(packetCount));
  display.drawHorizontalLine(0, 11, 128);
  snprintf(line, sizeof(line), "Roll : %7.2f deg", angleX);
  display.drawString(0, 14, line);
  snprintf(line, sizeof(line), "Pitch: %7.2f deg", angleY);
  display.drawString(0, 26, line);
  snprintf(line, sizeof(line), "Yaw  : %7.2f deg", angleZ);
  display.drawString(0, 38, line);
  snprintf(line, sizeof(line), "T:%.1fC  RSSI:%d", temperature, rssi);
  display.drawString(0, 52, line);
}

// ── OLED: Accelerometer page ──────────────────────────────────
void drawAccelPage() {
  char line[28];
  display.setFont(ArialMT_Plain_10);
  display.drawString(0, 0, "ACCELEROMETER");
  display.drawHorizontalLine(0, 11, 128);
  snprintf(line, sizeof(line), "X: %7.3f g", accX);
  display.drawString(0, 18, line);
  snprintf(line, sizeof(line), "Y: %7.3f g", accY);
  display.drawString(0, 33, line);
  snprintf(line, sizeof(line), "Z: %7.3f g", accZ);
  display.drawString(0, 48, line);
}

// ── OLED: Gyroscope page ──────────────────────────────────────
void drawGyroPage() {
  char line[28];
  display.setFont(ArialMT_Plain_10);
  display.drawString(0, 0, "GYROSCOPE");
  display.drawHorizontalLine(0, 11, 128);
  snprintf(line, sizeof(line), "X: %7.2f d/s", gyroX);
  display.drawString(0, 18, line);
  snprintf(line, sizeof(line), "Y: %7.2f d/s", gyroY);
  display.drawString(0, 33, line);
  snprintf(line, sizeof(line), "Z: %7.2f d/s", gyroZ);
  display.drawString(0, 48, line);
}

// ── Page dots ─────────────────────────────────────────────────
void drawPageDots() {
  for (uint8_t i = 0; i < 3; i++) {
    int x = 108 + i * 8;
    if (i == displayPage) display.fillRect(x, 0, 5, 5);
    else                  display.drawRect(x, 0, 5, 5);
  }
}

// ── Update OLED ───────────────────────────────────────────────
void updateOLED() {
  if (millis() - lastPageSwitch > PAGE_INTERVAL_MS) {
    displayPage    = (displayPage + 1) % 3;
    lastPageSwitch = millis();
  }

  display.clear();

  // Show "NO SIGNAL" if no packet received recently
  if (isStale()) {
    display.setFont(ArialMT_Plain_16);
    display.drawString(10, 18, "NO SIGNAL");
    display.setFont(ArialMT_Plain_10);
    display.drawString(10, 40, "Waiting for sender...");
    display.display();
    return;
  }

  drawPageDots();

  switch (displayPage) {
    case 0: drawAnglesPage(); break;
    case 1: drawAccelPage();  break;
    case 2: drawGyroPage();   break;
  }

  display.display();
}

// ─────────────────────────────────────────────────────────────
void loop() {
  receiveLoRa();
  updateOLED();
}
