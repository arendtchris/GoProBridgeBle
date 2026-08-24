/*
 * ESP32-C3  ↔  Betaflight  MSP Bridge
 * Modular: msp.h / msp.cpp
 * - Bidirektional
 * - Sauberer Frame-Parser (v1 + v2)
 * - Custom-OSD-Messages
 * - Debug Incoming-Stream
 * - Kein doppeltes MSP::MSP() / begin() / setCustomMessage()
 */

#include "msp.h"
#include "Camera.h"
#include "CommandParser.h"

HardwareSerial MSPSerial(1);  // UART1
MSP msp;                      // einziges MSP-Objekt


Camera camera;
CommandParser parser;

// Optionaler Callback für fertige Frames
void onMspFrame(const MspFrame& f) {
  // Beispiel: auf bestimmte Commands reagieren
  // if (f.cmd == 101 && f.valid) { ... }
}

bool cameraReady = false;

void setup() {
  Serial.begin(115200);
  delay(400);

  // NimBLE global initialisieren
  NimBLEDevice::init("");
  NimBLEDevice::setSecurityAuth(true, true, true);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);

  msp.begin(MSPSerial, MSP_RX_PIN, MSP_TX_PIN, MSP_BAUD);

  msp.onFrame(onMspFrame);

  delay(100);
  msp.sendV1(1);  // API_VERSION

  Serial.println("\n=== ESP32-C3 MSP Bridge ===");
  if (!camera.scan(5000)) {
    Serial.println("Scan fehlgeschlagen");
    return;
  }

  if (!camera.connect()) {
    Serial.println("Connect fehlgeschlagen");
    return;
  }

  cameraReady = true;
}



void loop() {
  // Non-blocking Parser + Debug
  msp.update();

  if (!cameraReady) return;

  // Reconnect bei Verbindungsverlust
  if (!camera.isConnected()) {
    Serial.println("Verbindung verloren – versuche Reconnect...");
    if (camera.connect()) {
      Serial.println("Reconnect erfolgreich");
    } else {
      Serial.println("Reconnect fehlgeschlagen, warte 5s...");
      delay(5000);
    }
    return;
  }

  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    Serial.println(cmd);
    parser.handle(camera,msp, cmd);
  }

  // ----- Custom-OSD alle 1 Sekunde -----
  static uint32_t lastOsd = 0;
  if (millis() - lastOsd >= 1000) {
    lastOsd = millis();

    msp.sendCustomOsd(0, "Rec On");
    msp.sendCustomOsd(1, "Bat 50%");
    msp.sendCustomOsd(2, "Min 111.89");
    msp.sendCustomOsd(3, "Resolution 4k");
 //   msp.sendV1(101);  // MSP_STATUS
   // msp.sendV1(105);  // MSP_RC
  }
}