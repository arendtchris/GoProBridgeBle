#include "Camera.h"

Camera camera;

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n=== GoPro Camera Class Demo ===");

  // NimBLE global initialisieren
  NimBLEDevice::init("");
  NimBLEDevice::setSecurityAuth(true, true, true);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);

  if (!camera.scan(5000)) {
    Serial.println("Scan fehlgeschlagen");
    return;
  }

  if (!camera.connect()) {
    Serial.println("Connect fehlgeschlagen");
    return;
  }

  camera.printChannels();

  // Test
  camera.queryBattery();
  delay(800);

  if (camera.shutter(true)) {
    Serial.println("Aufnahme läuft...");
    delay(4000);
    camera.shutter(false);
    Serial.println("Aufnahme gestoppt");
  }
}

void loop() {
  // später Keep-Alive etc.
}